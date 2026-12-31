    case 105:
        if(d&0x400){
            if(s==front||(front&&s==front->back))clearVideoState();
            if(s==target&&gpuScene()){int rect[]={0,0,s->w,s->h};clearArea(a?P(a):rect,1,0,1);}
            else if(s&&s->pixels){
                int *dr=P(a);
                int x0=dr?clampi(dr[0],0,(int)s->w):0,y0=dr?clampi(dr[1],0,(int)s->h):0;
                int x1=dr?clampi(dr[2],0,(int)s->w):(int)s->w,y1=dr?clampi(dr[3],0,(int)s->h):(int)s->h;
                W fill=r[6]?(W)A(r[6])[20]:0;
                for(int y=y0;y<y1;y++)for(int x=x0;x<x1;x++)s->pixels[y*s->w+x]=fill;
                s->sent=0;
                if(s==front)present(s);
            }
        }else if(b){
            Surf *src=P(b);int *dr=P(a),*sr=P(c);
            bitcopy(s,dr?dr[0]:0,dr?dr[1]:0,sr?sr[2]-sr[0]:src->w,sr?sr[3]-sr[1]:src->h,src,sr?sr[0]:0,sr?sr[1]:0);
            if(s==front){
                if(src==s->back&&gpuScene())memset(src->pixels,0,src->w*src->h*2);
                present(s);
            }
        }
        break;
    case 117:V(a)=self;break;
    case 129:s->sent=0;s->keyed=b!=0;if(b)s->key=V(b);break;
    case 324:if(a==1)material=P(b);else if(a==2)ambient=b;break;
    case 325:if(a<=3){memcpy(transform+a,P(b),64);dirty=1;}break;
    case 326:if(a<=3)memcpy(P(b),transform+a,64);break;
    case 327:if(a<=3){transform[a]=multiply(*(Matrix*)b,transform[a]);dirty=1;}break;
    case 328:drawList(a,b,P(c),d,NULL,d);break;
    case 329:drawList(a,b,P(c),d,P(r[6]),r[7]);break;
    case 334:case 335:{
        VB *v=P(b);
        taggedShip=v->ship;
        if(method==335)drawList(a,v->desc[2],v->data,v->desc[3],P(c),d);
        else if(c+d<=v->desc[3])drawList(a,v->desc[2],v->data+32*c,d,NULL,d);
        taggedShip=0;break;}
    case 338:if(!a)tex=b?((Surf*)b)->back:NULL;break;
    case 339:if(b<32)V(c)=stageState[b];break;
    case 340:if(!a&&b<32)stageState[b]=c;break;
    case 406:projectBounds(a,A(b),c,P(d));break;
    case 413:for(int j=0;j<16;j++)if(!lights[j]){lights[j]=P(a);break;}break;
    case 414:for(int j=0;j<16;j++)if(lights[j]==P(a))lights[j]=NULL;break;
    case 416:memcpy(P(a),&view,sizeof(view));break;
    case 417:if(A(a)[1]+A(a)[3]<=800 && A(a)[2]+A(a)[4]<=600 && A(a)[3] && A(a)[4])memcpy(&view,P(a),sizeof(view));break;
    case 420:for(U i=0;i<a;i++)clearArea((int*)b+4*i,c,d,*(float*)(r+6));break;
    case 603:memcpy(A(self)+2,P(a),80);break;
    case 604:memcpy(P(a),A(self)+2,80);break;
    case 605:V(b)=self;break;
    case 705:
        processVB((VB*)s,b,c,P(d),r[6]);
        ((VB*)s)->ship=identifyShip();
        break;
